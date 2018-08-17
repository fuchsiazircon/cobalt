library(glmnet)

## define a simple struct to store linear system data
LinSystem <- function(A, x, name) {
  LinSystem <- list(A = A, x = x, name = name, beta = 0, lambda = 0)
  
  class(LinSystem) <- append(class(LinSystem),"LinSystem")
  return (LinSystem)
}

## small matrices testing 0.0
## nonsingular (square invertible) binary matrix
A_inv <- matrix(c(1, 0, 0, 1, 0, 0, 1, 0, 0, 1,
                 0, 1, 0, 0, 1, 0, 0, 1, 0, 0,
                 0, 0, 1, 0, 0, 1, 0, 0, 1, 0,
                 0, 0, 0, 1, 0, 0, 1, 0, 0, 1,
                 0, 0, 0, 0, 1, 0, 0, 1, 0, 0,
                 0, 0, 0, 0, 0, 1, 0, 0, 1, 0,
                 0, 0, 0, 0, 0, 0, 1, 0, 0, 1,
                 0, 0, 0, 0, 0, 0, 0, 1, 0, 0,
                 0, 0, 0, 0, 0, 0, 0, 0, 1, 0,
                 0, 0, 0, 0, 0, 0, 0, 0, 0, 1), 
              nrow = 10, ncol = 10, byrow = TRUE)


## overdetermined binary matrix 
A_overdet <- matrix(c(1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 1, 0,
                     0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 1,
                     0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0,
                     0, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1,
                     0, 0, 0, 0, 1, 0, 0, 1, 0, 0, 0, 1, 0,
                     0, 0, 0, 0, 0, 1, 0, 0, 1, 0, 1, 0, 0,
                     0, 0, 0, 0, 0, 0, 1, 0, 0, 1, 0, 0, 1,
                     0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0,
                     0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 1, 0,
                     0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0), 
                   nrow = 10, ncol = 13, byrow = TRUE)

## underdetermined binary matrix 
A_underdet <- matrix(c(1, 0, 0, 1, 0, 0, 1, 0, 
                      0, 1, 0, 0, 1, 0, 0, 1, 
                      0, 0, 1, 1, 0, 1, 1, 0, 
                      0, 0, 0, 1, 0, 0, 1, 0, 
                      0, 0, 0, 0, 1, 0, 0, 1, 
                      0, 0, 0, 0, 0, 1, 0, 0,
                      0, 0, 0, 0, 0, 0, 1, 0, 
                      0, 0, 0, 0, 0, 0, 0, 1,
                      0, 0, 0, 1, 0, 0, 1, 0,
                      0, 0, 0, 1, 1, 0, 0, 0), 
                   nrow = 10, ncol = 8, byrow = TRUE)

## ill-conditioned matrix
A_illcond = matrix(c(1, 0, 0, 0, 0, 0, 0, 0, 0, 3^10,
                     0, 1, 0, 0, 0, 0, 0, 0, 0, 3^9,
                     0, 0, 1, 0, 0, 0, 0, 0, 0, 3^8,
                     0, 0, 0, 1, 0, 0, 0, 0, 0, 3^7,
                     0, 0, 0, 0, 1, 0, 0, 0, 0, 3^6,
                     0, 0, 0, 0, 0, 1, 0, 0, 0, 3^5,
                     0, 0, 0, 0, 0, 0, 1, 0, 0, 3^4,
                     0, 0, 0, 0, 0, 0, 0, 1, 0, 3^3,
                     0, 0, 0, 0, 0, 0, 0, 0, 1, 3^2,
                     0, 0, 0, 0, 0, 0, 0, 0, 0, 1), 
                  nrow = 10, ncol = 10, byrow = TRUE)
condn <- kappa(A_illcond)

x1 = c(1,15,-1,100,1,10,-1,2,200,50)
x2 = c(1,15,-1,100,1,10,-1,2,200,50,0,35,-5)
x3 = c(1,15,-1,100,1,10,-1,200)
x4 = c(1,15,-1,100,1,10,-1,2,200,50)

systems <- list( LinSystem(A_inv, x1, 'invertible'), 
                 LinSystem(A_overdet, x2, 'overdetermined'), 
                 LinSystem(A_underdet, x3, 'underdetermied'),
                 LinSystem(A_illcond, x4, 'ill-conditioned') )

lambda_path = c(10, 5.0, 1.0, 0.5, 0.25, 0.1, 0.05, 0.01)
i = 1
for (sys in systems) {
  y = sys$A %*% sys$x
  # try pure lasso with a path of penalty coefficients
  run <- glmnet(sys$A , y, family = "gaussian", alpha = 1.0, 
                                          lambda = lambda_path, standardize = FALSE,
                                          intercept = FALSE)
  sys$beta <- run$beta
  sys$lambda <- run$lambda
  systems[[i]] <- sys # need to go around that
  i <- i + 1
}



